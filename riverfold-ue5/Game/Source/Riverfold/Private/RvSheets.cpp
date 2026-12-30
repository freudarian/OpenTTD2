/* Draws the windows that the library Ui describes, and passes on the clicks. One function for each kind of part draws every window. See Docs/windows.md. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "rvart/icon.h"
#include "rvui/music.h"
#include "rvui/own_music.h"
#include "rvui/style.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

/* The colours of these windows, all here, so that they are easy to change. */
namespace
{
	const FLinearColor UiBack(0.02f, 0.03f, 0.03f, 0.88f), UiInk(0.93f, 0.9f, 0.82f), UiDim(0.93f, 0.9f, 0.82f, 0.6f), UiGold(1, 0.68f, 0.25f), UiBad(1, 0.34f, 0.24f), UiGood(0.45f, 0.85f, 0.4f);
	const FLinearColor UiRow(1, 1, 1, 0.045f), UiOver(1, 1, 1, 0.12f), UiPicked(1, 0.68f, 0.25f, 0.28f), UiBar(0.45f, 0.85f, 0.4f, 0.22f), UiShade(0, 0, 0, 0.5f);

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
/** "1935" in "It is made from 1935". Empty: no year in it. */
static FString YearIn(const std::string& Text)
{
	for (size_t i = 0; i + 4 <= Text.size(); i++)
	{
		size_t N = 0;
		while (i + N < Text.size() && std::isdigit(static_cast<unsigned char>(Text[i + N]))) N++;
		if (N == 4) return Words(Text.substr(i, 4));
		i += N;
	}
	return FString();
}
int32 RvIconNumber(const char* Name) { return IconNumber(Name); }

rvui::Ask ARvPlayer::Who() const
{
	rvui::Ask Me;
	Me.company = 1; Me.player = 1;
	Me.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	return Me;
}

/** A button of the bottom bar: the bar for one kind of transport opens, or closes when it was open. */
void ARvPlayer::OpenBar(int32 Which)
{
	if (Which < 0 || Which >= int32(rvui::Bars().size())) return;
	ChooseTool(RvLook);
	if (bHand) DropHand();
	Sheet = RvNoSheet;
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
	if (!HasHand()) { Seen = rvui::Preview(); SeenKey = 0; }
	bUi = Panes.Num() > 0;
}


void ARvPlayer::SendUi(int32 Index)
{
	if (!Panes.IsValidIndex(Index)) return;
	rvui::Ask& Ask = Panes[Index].Ask;
	Ask.company = 1; Ask.player = 1;
	Ask.eye = {Focus.X, Focus.Y};
	Ask.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	if (Panes[Index].bShelf) { World->WantSheet(nullptr, Panes[Index].Slot); Panes[Index].Own = RvShelfSheet(Ask); return; } // It changes only by a click.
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

/** Opens a window, or changes the one that the click came from. A window that is open already comes to the front. */
void ARvPlayer::OpenUi(const rvui::Ask& Wanted, int32 From, bool bInPlace, bool bShelf)
{
	rvui::Ask Ask = Wanted;
	/* The languages always come from the shelf, and a window of the shelf stays one. */
	const bool bSame = Panes.IsValidIndex(From) && Panes[From].bShelf && Panes[From].Ask.window == Ask.window;
	bShelf |= bSame || Ask.window == rvui::Window::Languages;
	if (bShelf) ShelfChoice(Ask, bSame);
	if (Ask.window == rvui::Window::News) KeepNews(&Ask, !Panes.IsValidIndex(From) || Panes[From].Ask.window != Ask.window);
	if (From == -1) { ChooseTool(RvLook); Sheet = RvNoSheet; } // The map stays open beside it.
	if (Ask.window == rvui::Window::Vehicle && Ask.about && Ask.about != Chosen) { Chosen = Ask.about; bFollow = false; } // The camera follows the one that was looked at last.
	if (rvui::IsTool(Ask.window))
	{
		/* A tool in the hand: its window holds the options. Other options keep what was begun. */
		rvui::Ask Mine = Ask; Mine.company = 1; Mine.player = 1; Mine.taste = std::make_shared<const rvui::Taste>(GRvTaste);
		if (!bHand) ChooseTool(RvLook);
		if (Bench.hand) { while (Bench.hand && Bench.Cancel()) {} SyncBench(); }
		if (bHand && Hand.ask.window == Mine.window) Hand.ask = Mine; else Hand = World->TakeHand(Mine);
		bHand = true; bHandDown = bHandWas = false; HandWait = 0;
		int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bTool; });
		if (Index < 0) { FPane New; New.bTool = true; New.Slot = RV_PANES - 1; New.At = FVector2D(-1, -1); Index = Panes.Add(New); }
		Panes[Index].Ask = Hand.ask;
		bUi = true;
		SendUi(FrontPane(Index));
		return;
	}
	if (Panes.IsValidIndex(From) && !Panes[From].bTool && !Panes[From].bBar && (bInPlace || Panes[From].Ask.window == Ask.window)) { Panes[From].Ask = Ask; Panes[From].bShelf = bShelf; SendUi(From); return; }
	for (int32 i = 0; i < Panes.Num(); i++) if (!Panes[i].bTool && !Panes[i].bBar && Panes[i].bShelf == bShelf && Panes[i].Ask.window == Ask.window && Panes[i].Ask.about == Ask.about && Panes[i].Ask.kind == Ask.kind && (Ask.window != rvui::Window::View || Ask.about || Panes[i].Ask.filter == Ask.filter)) { Panes[i].Ask = Ask; SendUi(FrontPane(i)); return; }
	/* The last place is for a tool. When all others are taken, the oldest window goes. */
	auto Count = [this] { int32 N = 0; for (const FPane& P : Panes) N += !P.bTool && !P.bBar; return N; };
	while (Count() >= RV_PANES - 2) ClosePane(Panes.IndexOfByPredicate([](const FPane& P) { return !P.bTool && !P.bBar; }));
	FPane New;
	New.Ask = Ask; New.bShelf = bShelf;
	for (int32 Slot = 0; Slot < RV_PANES - 2; Slot++) if (PaneOf(Slot) < 0) { New.Slot = Slot; break; }
	New.At = FVector2D(-1, -1); // The first drawing gives it a place.
	Panes.Add(New);
	bUi = true;
	SendUi(Panes.Num() - 1);
}

void ARvPlayer::ClosePane(int32 Index)
{
	if (!Panes.IsValidIndex(Index)) return;
	if (bUiAsked && UiAskedSlot == Panes[Index].Slot) bUiAsked = false;
	if (Panes[Index].bTool) bHand = false;
	if (UiDrag == Panes[Index].Slot) UiDrag = -1;
	World->WantSheet(nullptr, Panes[Index].Slot);
	Panes.RemoveAt(Index);
	bUi = Panes.Num() > 0;
}

void ARvPlayer::CloseUi()
{
	while (Bench.Cancel()) {}
	while (Panes.Num()) ClosePane(Panes.Num() - 1);
	Seen = rvui::Preview(); SeenKey = 0;
	bUi = false; bUiAsked = false; bHand = false;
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
	if (Panes.Num()) { ClosePane(Panes.Num() - 1); return true; }
	return false;
}

/** A tool of the library Ui in the hand. It looks at the mouse ten times in a second, and at once when the button goes down or up. */
void ARvPlayer::UseHand(float Delta, bool bOver, const FVector& At, bool bHit, bool bDown, bool bOther)
{
	if (!HasHand()) return;
	HandWait += Delta;
	auto Look = [&](bool bPressed) {
		const bool bOfBar = Bench.hand.has_value();
		rvui::Mouse Now;
		Now.at = {At.X, At.Y}; Now.over = bOver && !OnMap(); Now.down = bPressed; Now.far = Distance; Now.seconds = HandWait; Now.other = bOther;
		HandWait = 0;
		rvui::Reply R = World->UseHand(bOfBar ? *Bench.hand : Hand, Now);
		if (bOfBar) Bench.hand = R.hand; else Hand = R.hand;
		const int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bTool; });
		const int32 Slot = Index >= 0 ? Panes[Index].Slot : -1;
		if (!R.say.empty()) Tell(Words(R.say), false);
		if (!R.act.Nothing())
		{
			/* What a tool of a bar builds: the bench hears how it went, and other windows open beside the bar. */
			const bool bOk = DoUi(R.act, bOfBar ? -1 : Slot);
			if (bOfBar && !R.act.commands.empty()) { BenchDone += bOk; World->WithWorld([&](const rv::World& W) { Bench.Built(W, bOk); }); SyncBench(); }
		}
		if (R.ask && HasHand()) { UiAsked = *R.ask; UiAskedSlot = Slot; bUiAsked = true; UiTyped = Words(UiAsked.input.text); UiNumber = UiAsked.input.number; UiArea.clear(); }
		/* What a click would do now, when that may have changed. */
		if (HasHand()) World->WithWorld([&](const rv::World& W) {
			const rvui::Thought T = rvui::Think(W, Bench.hand ? *Bench.hand : Hand);
			if (T.key == SeenKey) return;
			SeenKey = T.key;
			Seen = T ? T.work(W.land) : rvui::Preview();
		});
	};
	/* A short click can go down and up within one frame: the tool sees both. */
	if (bHit && bOver && !bHandDown) { bHandDown = true; Look(true); }
	if (HasHand() && bHandDown && !bDown) { bHandDown = false; Look(false); }
	else if (HasHand() && HandWait >= 0.1) Look(bHandDown);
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
		bool bTaken = false;
		World->WithWorld([&](const rv::World& W) { bTaken = Bench.Click(W, Act, bInBar); });
		if (bTaken) { SyncBench(); return true; }
		const bool bOk = DoUi(Act, -1); // Undo, or another window: as everywhere, and it opens beside the bar.
		SyncBench();
		return bOk;
	}
	if (Act.run) World->Loop(); // Waits for the step: what runs here can be about the GameLoop itself.
	if (Act.run) if (const std::string Wrong = Act.run(); !Wrong.empty()) { Tell(Words(Wrong), false); return false; }
	bool bOk = true;
	FString Told;
	uint32 Made = 0;
	const bool bShelf = Panes.IsValidIndex(PaneOf(Slot)) && Panes[PaneOf(Slot)].bShelf; // Rules of the next game: no world hears of them.
	for (const rv::Command& C : Act.commands)
	{
		const rv::Result R = bShelf ? ShelfDo(C) : World->Do(C.what);
		if (R.ok) { Made = R.id; if (!R.message.empty()) Told = Words(R.message); continue; }
		if (bOk) Told = Words(R.message);
		bOk = false;
		if (!Act.each) break;
	}
	/* More commands for what was just made: a new point goes into the orders this way. */
	if (bOk && Act.with_new) for (const rv::Command& C : Act.with_new(Made))
	{
		const rv::Result R = World->Do(C.what);
		if (R.ok) { if (!R.message.empty()) Told = Words(R.message); continue; }
		Told = Words(R.message); bOk = false;
		break;
	}
	/* Another look for a station: only the picture shows it, so it has to be made again. */
	if (bOk) for (const rv::Command& C : Act.commands) if (const auto* What = std::get_if<rv::StationCommand>(&C.what)) if (const auto* Look = std::get_if<rv::SetStyle>(What))
		if (const auto& Infos = World->Now().Infos) if (const FRvStationInfo* I = Infos->Stations.FindByPredicate([&](const FRvStationInfo& S) { return S.Id == Look->station; })) World->Redraw(I->Place, 400);
	if (!bOk) { if (!Act.quiet) Tell(Told.IsEmpty() ? TEXT("That is not possible") : Told, false); }
	else if (!Told.IsEmpty()) Tell(Told, true);
	else if (!Act.done.empty()) Tell(Words(Act.done), true);
	if (Act.keep && Act.keep->what == rvui::Keep::What::AddOnList) { const FString Why = RvKeepList(*Act.keep); Tell(Why.IsEmpty() ? TEXT("The list is kept") : Why, Why.IsEmpty()); }
	else if (Act.keep) Tell(TEXT("Keeping this in a file comes in a later version"), false);
	if (Act.taste)
	{
		/* What the player likes, at once, and kept in the settings file. The songs in the folder are not a choice. */
		const auto Mine = GRvTaste.mine;
		GRvTaste = *Act.taste; GRvTaste.mine = Mine;
		for (int32 i = 0; i < 5; i++) GRvLoud[i + 1] = GRvTaste.loud[i];
		RvKeepLoud(true);
		World->Loop().Likes(GRvTaste);
		Bench.Remember(GRvTaste);
	}
	rvui::Carry(RvJukebox(), Act);
	if (Act.shoot) TakePicture(*Act.shoot);
	if (Act.open_music) FPlatformProcess::ExploreFolder(RvOwnMusic()->Folder().c_str());
	if (bOk || Act.each)
	{
		if (Act.go)
		{
			rvui::Ask Next = *Act.go;
			if (Act.about_new) Next.about = Made;
			if (Next.window == rvui::Window::Map) { ShowMap(true, &Next); return bOk; } // Beside this window, which stays.
			const int32 From = PaneOf(Slot);
			OpenUi(Next, From < 0 ? -2 : From, bInPlace); // -2: from a window that is gone, so the tools of the game stay as they are.
		}
		if (Act.look)
		{
			GoTo(FVector2D(Act.look->p.x, Act.look->p.y), Act.look->far);
			if (Act.look->follow) { Chosen = Act.look->follow; bFollow = true; }
		}
		if (Act.close) { ClosePane(PaneOf(Slot)); return bOk; }
	}
	SendUi(PaneOf(Slot));
	return bOk;
}

void ARvPlayer::PressUi(int32 Value)
{
	/* A click on a window brings it to the front, and a press on its head pulls it along. */
	if (Value <= -2000000) { if (const int32 Index = PaneOf(-2000000 - Value); Index >= 0) { UiDrag = Panes[Index].Slot; UiGrip = Mouse - Panes[Index].At; FrontPane(Index); } return; }
	if (Value <= -1000000) { FrontPane(PaneOf(-1000000 - Value)); return; }
	if (Value >= 0)
	{
		if (Value >= int32(UiActs.size())) return;
		const FUiAct Copy = UiActs[Value];
		FrontPane(PaneOf(Copy.Slot));
		DoUi(Copy.Act, Copy.Slot, Copy.bInPlace);
		return;
	}
	const int32 i = -Value - 1;
	if (i >= int32(UiNeeds.size())) return;
	UiAsked = UiNeeds[i].first;
	UiAskedSlot = UiNeeds[i].second;
	FrontPane(PaneOf(UiAskedSlot));
	bUiAsked = true;
	UiTyped = Words(UiAsked.input.text);
	UiNumber = UiAsked.input.number;
	UiArea.clear();
	if (OnMap() && !HasHand()) ChooseTool(RvLook);
}

/** An answer in the small window that asks for something. -1: no, -2: yes or ready, -3 and -4: less and more, from 0: that option. */
void ARvPlayer::GiveUi(int32 Value)
{
	if (!bUiAsked) return;
	const rvui::Input& In = UiAsked.input;
	if (Value == -3) { UiNumber = FMath::Max<int64>(In.least, UiNumber - FMath::Max<int64>(1, In.step)); return; }
	if (Value == -4) { UiNumber = FMath::Min<int64>(In.most, UiNumber + FMath::Max<int64>(1, In.step)); return; }
	bUiAsked = false;
	if (Value == -1) return;
	rvui::Given Given;
	Given.text = TCHAR_TO_UTF8(*UiTyped);
	Given.number = UiNumber;
	if (Value >= 0 && Value < int32(In.options.size())) { Given.number = In.options[Value].value; if (In.need == rvui::Need::Vehicle || In.need == rvui::Need::Station) Given.id = uint32(In.options[Value].value); }
	DoUi(UiAsked.Do(Given), UiAskedSlot);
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
	if (Sort == 0 || Sort == int32(rvui::Kind::Road)) for (const FRvRoadView& V : Now.Wheels) if (!V.bCar && V.Company == 1 && V.Holds.Num())
		if (const double Far = FVector2D::Distance(At, FVector2D(V.Holds[0] + V.Holds.Last()) / 2); Far < Near) { Near = Far; Found = V.Id; }
	if (Sort == 0 || Sort == int32(rvui::Kind::Ship)) for (const FRvShipView& V : Now.Ships) if (V.Company == 1)
		if (const double Far = FVector2D::Distance(At, V.P) - rv::ShipModels()[V.Model].length / 25.0; Far < Near) { Near = Far; Found = V.Id; }
	if (Sort == 0 || Sort == int32(rvui::Kind::Plane)) for (const FRvPlaneView& V : Now.Planes) if (V.Company == 1)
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
	DoUi(UiAsked.Do(Given), UiAskedSlot);
}

/** Letters for a field. True while a field is open: then no key does anything else. */
bool ARvPlayer::TypeUi(APlayerController* PC)
{
	if (!bUi || !bUiAsked || UiAsked.input.need != rvui::Need::Text) return false;
	static const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (UiTyped.Len() < 40)
	{
		for (TCHAR c = TEXT('A'); c <= TEXT('Z'); c++) if (PC->WasInputKeyJustPressed(FKey(FName(*FString::Chr(c))))) UiTyped.AppendChar(bShift ? c : FChar::ToLower(c));
		for (int32 i = 0; i < 10; i++) if (PC->WasInputKeyJustPressed(Digits[i])) UiTyped.AppendChar(TCHAR('0' + i));
		if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) UiTyped.AppendChar(TEXT(' '));
		if (PC->WasInputKeyJustPressed(EKeys::Hyphen)) UiTyped.AppendChar(TEXT('-'));
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && UiTyped.Len()) UiTyped.LeftChopInline(1);
	if (PC->WasInputKeyJustPressed(EKeys::Enter)) GiveUi(-2);
	else if (PC->WasInputKeyJustPressed(EKeys::Escape)) GiveUi(-1);
	return true;
}

UTexture2D* ARvHud::Choice(const char* Name)
{
	const FName Key(UTF8_TO_TCHAR(Name));
	if (const TObjectPtr<UTexture2D>* Found = Choices.Find(Key)) return Found->Get();
	const FString File = FPaths::ProjectContentDir() / TEXT("Choices") / Key.ToString() + TEXT(".png");
	UTexture2D* Made = FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
	Choices.Add(Key, Made);
	return Made;
}

static FLinearColor SeenColour(rvui::Tone Tone, uint8 Company)
{
	return Tone == rvui::Tone::Bad ? UiBad : Tone == rvui::Tone::Warning ? UiGold : Tone == rvui::Tone::Company ? RvPaintColour(Company) : Tone == rvui::Tone::Dim ? UiDim : Tone == rvui::Tone::Good ? UiGood : UiInk;
}

/** One mark over the land, drawn on the screen. */
void ARvHud::DrawMark(const ARvPlayer& P, const rvui::Mark& M, float S)
{
	UFont* Font = GEngine->GetMediumFont();
	auto Place = [&](const rv::Vec3& At, bool bHangs) { return Project(FVector(At.x, At.y, (bHangs ? At.z : P.World->Surface(At.x, At.y)) + 0.5) * 100); };
	const FLinearColor Is = SeenColour(M.tone, M.company);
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
	else if (M.shape != rvui::Mark::Shape::Spot)
	{
		/* A line is as thick on the screen as it is wide on the land, but never thinner than two points. */
		const bool bArea = M.shape == rvui::Mark::Shape::Area;
		float Thick = 2 * S;
		if (!bArea && N > 1)
		{
			const rv::Vec3& A = M.points[N / 2];
			const FVector Q0 = Place(A, M.hangs), Q1 = Place({A.x + M.wide, A.y, A.z}, M.hangs), Q2 = Place({A.x, A.y + M.wide, A.z}, M.hangs);
			if (Q0.Z > 0 && Q1.Z > 0 && Q2.Z > 0) Thick = FMath::Clamp(float(FMath::Max(FVector2D::Distance(FVector2D(Q0), FVector2D(Q1)), FVector2D::Distance(FVector2D(Q0), FVector2D(Q2)))) * 0.7f, 2 * S, 60 * S);
		}
		FVector Before = Place(M.points[0], M.hangs);
		for (int32 i = 1; i < N + (bArea ? 1 : 0); i++)
		{
			const FVector Q = Place(M.points[i % N], M.hangs);
			if (Q.Z > 0 && Before.Z > 0) AHUD::DrawLine(Before.X, Before.Y, Q.X, Q.Y, Thick > 4 * S ? Is.CopyWithNewOpacity(0.45f) : Is, Thick);
			Before = Q;
		}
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
		if (!M.text.empty()) { const FString Text = Said(M.text); float Tw = 0, Th = 0; GetTextSize(Text, Tw, Th, Font, 0.9f * S); DrawRect(UiBack, Tx - 3 * S, Q.Y - 28 * S, Tw + 6 * S, Th + 4 * S); WriteText(Text, Is, Tx, Q.Y - 26 * S, Font, 0.9f * S); }
	}
}

/** What a click with the tool in the hand would do: marks on the land, and beside the mouse what it is, the price, and why not. */
void ARvHud::DrawSeen(const ARvPlayer& P, float S)
{
	const rvui::Preview& Seen = P.Seen;
	if (!Seen.shown) return;
	for (const rvui::Mark& M : Seen.marks) DrawMark(P, M, S);
	if (Seen.where) if (const FVector Q = Project(FVector(Seen.where->x, Seen.where->y, Seen.where->z + 0.5) * 100); Q.Z > 0) { AHUD::DrawLine(Q.X - 9 * S, Q.Y - 9 * S, Q.X + 9 * S, Q.Y + 9 * S, UiBad, 3 * S); AHUD::DrawLine(Q.X - 9 * S, Q.Y + 9 * S, Q.X + 9 * S, Q.Y - 9 * S, UiBad, 3 * S); }
	DrawTip(P, Seen, S);
}

/** Beside the mouse: what it is, the price, the measurements, and why not. */
void ARvHud::DrawTip(const ARvPlayer& P, const rvui::Preview& Seen, float S)
{
	if (!Seen.shown) return;
	UFont* Font = GEngine->GetMediumFont();
	/* The words beside the mouse. They grow with their text, so that another language fits too. */
	float Mx = -1, My = -1;
	if (!GetOwningPlayerController()->GetMousePosition(Mx, My)) return;
	for (const ARvPlayer::FPane& Pane : P.Panes) if (Pane.Box.bIsValid && Pane.Box.IsInside(FVector2D(Mx, My))) return;
	const rvui::Part Panel = Seen.Panel();
	TArray<TPair<FString, FLinearColor>> Lines;
	if (!Panel.title.empty()) Lines.Add({Said(Panel.title), UiGold});
	for (const rvui::Row& Row : Panel.rows)
	{
		FString Text;
		rvui::Tone Tone = rvui::Tone::Normal;
		for (const rvui::Cell& C : Row.cells) if (!C.text.empty()) { Text += (Text.IsEmpty() ? TEXT("") : TEXT(":  ")) + Said(C.text); if (C.tone != rvui::Tone::Normal) Tone = C.tone; }
		/* A long reason goes on in the next line. */
		if (!Text.IsEmpty()) for (const FString& Piece : Wrap(Text, 440 * S, Font, 0.95f * S)) Lines.Add({Piece, SeenColour(Tone, 0)});
	}
	if (&Seen == &P.Seen && P.Bench.hand && P.Bench.hand->ask.window >= rvui::Window::PlaceDepot && P.Bench.hand->ask.window <= rvui::Window::PlaceAirport) Lines.Add({TEXT("Ctrl + scroll: turn, or the other side.  Right button: ready"), UiDim});
	if (!Lines.Num()) return;
	float Wide = 0, Th = 0;
	for (const auto& Line : Lines) { float Tw = 0; GetTextSize(Line.Key, Tw, Th, Font, 0.95f * S); Wide = FMath::Max(Wide, Tw); }
	const float Bw = Wide + 20 * S, Bh = Lines.Num() * 21 * S + 12 * S;
	const float Bx = FMath::Min(Mx + 26 * S, Canvas->ClipX - Bw - 6 * S), By = FMath::Min(My + 26 * S, Canvas->ClipY - Bh - 110 * S);
	DrawRect(UiBack, Bx, By, Bw, Bh);
	for (int32 i = 0; i < Lines.Num(); i++) WriteText(Lines[i].Key, Lines[i].Value, Bx + 10 * S, By + 7 * S + i * 21 * S, Font, 0.95f * S);
}

/** All open windows, the oldest first, and the question that waits for a click on the map. */
void ARvHud::DrawUi(ARvPlayer& P, float S)
{
	P.UiActs.clear(); P.UiNeeds.clear(); P.UiSpots.Reset();
	P.UiOver = -1;
	if (!P.bUi && !P.bUiAsked) return;
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	if (P.UiDrag >= 0)
	{
		const int32 Index = P.PaneOf(P.UiDrag);
		if (Index < 0 || !GetOwningPlayerController()->IsInputKeyDown(EKeys::LeftMouseButton)) P.UiDrag = -1;
		else P.Panes[Index].At = FVector2D(FMath::Clamp(Mx - float(P.UiGrip.X), -500 * S, Canvas->ClipX - 120 * S), FMath::Clamp(My - float(P.UiGrip.Y), 0.f, Canvas->ClipY - 60 * S));
	}
	if (P.HasHand()) DrawSeen(P, S);
	for (int32 Index = 0; Index < P.Panes.Num(); Index++) if (!DrawPane(P, S, Index)) return;
	/* The window under the mouse takes the wheel and keeps clicks from the land. Between two windows the land is free. */
	for (const ARvPlayer::FPane& Pane : P.Panes) if (Pane.Box.bIsValid && (Pane.Box.IsInside(FVector2D(Mx, My)) || P.UiOver < 0))
	{
		if (!P.Window.bIsValid || Pane.Box.IsInside(FVector2D(Mx, My))) P.Window = Pane.Box;
		if (Pane.Box.IsInside(FVector2D(Mx, My))) P.UiOver = Pane.Slot;
	}
	if (!P.OnMap()) return;
	/* A question that a click on the map answers: a line at the top, and the choices that it has beside it. */
	UFont* Font = GEngine->GetMediumFont();
	const rvui::Input& In = P.UiAsked.input;
	FString Question = In.question.empty() ? Said(P.UiAsked.tip) : Said(In.question);
	if (In.need == rvui::Need::Area) Question += TEXT("   (") + RvSay(FString::Printf(TEXT("%d corners; click on the first one to close it"), int32(P.UiArea.size()))) + TEXT(")");
	float Tw = 0, Th = 0;
	GetTextSize(Question, Tw, Th, Font, 1.05f * S);
	const int32 Count = FMath::Min(int32(In.options.size()), 12);
	const float Bw = FMath::Max(Tw + 150 * S, 420 * S), Bh = (54 + (Count ? 30 + ((Count + 2) / 3) * 28 : 0)) * S, Bx0 = (Canvas->ClipX - Bw) / 2, By0 = 118 * S;
	DrawRect(UiBack.CopyWithNewOpacity(0.95f), Bx0, By0, Bw, Bh);
	DrawRect(UiGold, Bx0, By0, Bw, 2 * S);
	P.Buttons.Add({FBox2D(FVector2D(Bx0, By0), FVector2D(Bx0 + Bw, By0 + Bh)), ERvAct::Ui, -1000000 - RV_PANES});
	WriteText(Question, UiGold, Bx0 + 14 * S, By0 + 12 * S, Font, 1.05f * S);
	float Cx = Bx0 + Bw - 110 * S;
	Button(P, TEXT("Cancel"), Cx, By0 + 9 * S, S, ERvAct::UiGive, -1, false, true);
	if (Count) WriteText(TEXT("Click on the map, or choose:"), UiDim, Bx0 + 14 * S, By0 + 42 * S, Font, 0.9f * S);
	for (int32 i = 0; i < Count; i++)
	{
		const rvui::Option& O = In.options[i];
		float Ox = Bx0 + 14 * S + (i % 3) * (Bw - 28 * S) / 3;
		Button(P, O.text.empty() ? FString::Printf(TEXT("%lld"), (long long)O.value) : Said(O.text).Left(22), Ox, By0 + (66 + (i / 3) * 28) * S, S, ERvAct::UiGive, i, O.now, O.enabled);
	}
}

bool ARvHud::DrawPane(ARvPlayer& P, float S, int32 Index)
{
	bool bFresh = false;
	const int32 Slot = P.Panes[Index].Slot;
	const TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Held = P.Panes[Index].bShelf ? P.Panes[Index].Own : P.World->UiSheet(bFresh, Slot);
	bFresh |= P.Panes[Index].bShelf;
	if (!Held) return true;
	const rvui::Sheet& Sheet = *Held;
	if (Sheet.gone) { if (Sheet.back && !P.Panes[Index].bTool) P.OpenUi(*Sheet.back, Index, true); else P.ClosePane(Index); return false; }
	ARvPlayer::FPane& Pane = P.Panes[Index];
	if (bFresh) Pane.Ask.from = Sheet.from;
	UFont* Font = GEngine->GetMediumFont();
	/* Each new window opens a little to the right of and below the one before. A tool stands at the right side. */
	const float W = (Pane.bBar ? 620 : Pane.bTool ? 560 : 780) * S;
	/* The small window of a tool stands beside its bar, at the left of it. */
	FVector2D ToolPlace(Canvas->ClipX - W - 14 * S, 110 * S);
	for (const ARvPlayer::FPane& Each : P.Panes) if (Each.bBar && Each.At.X >= 0) ToolPlace = FVector2D(FMath::Max(6.0 * S, Each.At.X - W - 8 * S), Each.At.Y);
	if (Pane.At.X < 0) Pane.At = Pane.bShelf && P.Sheet == RvNew ? FVector2D(668 * S, 52 * S) /* Beside the window for a new game. */ : Pane.bBar ? FVector2D(Canvas->ClipX - W - 14 * S, 70 * S) : Pane.bTool ? ToolPlace : FVector2D((14 + (Slot % 5) * 44) * S, (52 + (Slot % 5) * 36) * S);
	const float Left = Pane.At.X, X = Left + 14 * S, Top = Pane.At.Y, Right = Left + W - 14 * S, Line = 24 * S;
	const float Floor = Canvas->ClipY - 100 * S;
	float& High = Pane.High;
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	const FVector2D Mouse(Mx, My);
	/* While the small window asks something, nothing below it listens. And a window under another one does not feel the mouse there. */
	bool bCovered = false;
	for (int32 i = Index + 1; i < P.Panes.Num(); i++) bCovered |= P.Panes[i].Box.bIsValid && P.Panes[i].Box.IsInside(Mouse);
	const bool bFree = !P.bUiAsked || P.OnMap();
	Pane.Box = FBox2D(FVector2D(Left, Top), FVector2D(Left + W, Top + High));
	P.Buttons.Add({Pane.Box, ERvAct::Ui, -1000000 - Slot});
	/* For dragging: what lies where. The window itself lies below all that is in it. */
	auto Lies = [&](const FBox2D& Box, uint64 Row, uint64 Cell, int32 Id = 0, bool bButton = false) { rvui::Spot Is; Is.row = Row; Is.cell = Cell; Is.button = Id; P.UiSpots.Add({Box, Slot, Is, bButton}); };
	Lies(Pane.Box, rvui::NO_ROW, 0);
	P.Buttons.Add({FBox2D(FVector2D(Left, Top), FVector2D(Left + W - 110 * S, Top + 34 * S)), ERvAct::Ui, -2000000 - Slot});
	DrawRect(UiBack.CopyWithNewOpacity(0.94f), Left, Top, W, High);
	DrawRect(Index == P.Panes.Num() - 1 ? UiGold.CopyWithNewOpacity(0.5f) : UiDim.CopyWithNewOpacity(0.2f), Left, Top + High - 1 * S, W, 1 * S);
	if (Sheet.company) DrawRect(RvPaintColour(Sheet.company), Left, Top, W, 3 * S);
	float Y = Top + 9 * S;
	const FVector2D Seen = bCovered ? FVector2D(-10000, -10000) : Mouse;

	auto Keep = [&](const rvui::Act& Act, bool bInPlace = false) { P.UiActs.push_back({Act, Slot, bInPlace}); return int32(P.UiActs.size()) - 1; };
	auto Colour = [&](rvui::Tone Tone, uint8 Company) {
		switch (Tone)
		{
			case rvui::Tone::Dim: return UiDim;
			case rvui::Tone::Title: case rvui::Tone::Warning: return UiGold;
			case rvui::Tone::Good: return UiGood;
			case rvui::Tone::Bad: return UiBad;
			case rvui::Tone::Company: return RvPaintColour(Company);
			default: return UiInk;
		}
	};
	auto Wide = [&](const FString& Text, float Size = 1) { float Tw = 0, Th = 0; GetTextSize(Text, Tw, Th, Font, Size * S); return Tw; };
	/* The key that does the same, small in the corner of the picture. A long one stands in the tip only. */
	auto KeyFor = [&](const rvui::Button& B, float Kx, float Ky) {
		if (B.key.empty() || B.key.size() > 3) return;
		const FString Key = RvAsIs(Words(B.key));
		DrawRect(UiBack.CopyWithNewOpacity(0.75f), Kx, Ky, Wide(Key, 0.7f) + 5 * S, 13 * S);
		WriteText(Key, UiInk, Kx + 2.5f * S, Ky, Font, 0.7f * S);
	};
	/* One button, of any shape. */
	auto Press = [&](const rvui::Button& B, float& Bx, float By, bool bInRow = false) {
		int32 Value = 0;
		if (B.input.need != rvui::Need::Nothing) { P.UiNeeds.push_back({B, Slot}); Value = -int32(P.UiNeeds.size()); }
		else Value = Keep(B.act);
		FString Label = Said(B.text);
		if (B.shape == rvui::Shape::Field) Label = B.input.text.empty() ? (Label.IsEmpty() ? FString(TEXT("Search...")) : Label) : RvAsIs(TEXT("\"") + Words(B.input.text) + TEXT("\""));
		if (B.input.need == rvui::Need::Pick) for (const rvui::Option& O : B.input.options) if (O.now && !O.text.empty()) Label = Said(O.text); // What is chosen now says more than the name of the menu.
		if (B.input.need == rvui::Need::Number && B.shape == rvui::Shape::Slider) Label += FString::Printf(TEXT(" %lld"), (long long)B.input.number);
		const FString Tip = Said(B.tip) + (B.enabled || B.why.empty() ? FString() : TEXT("  (") + Said(B.why) + TEXT(")")) + (B.key.empty() ? FString() : RvAsIs(TEXT("   [") + Words(B.key) + TEXT("]")));
		const int32 Picture = IconNumber(B.icon);
		const float From = Bx;
		const int32 Before = P.Buttons.Num();
		if (B.picture && *B.picture)
		{
			/* A choice with a picture: large, with its name below it. Without a file of that name, the icon large. */
			const float Pw = 124 * S, Ph = 93 * S;
			const FBox2D Box(FVector2D(Bx, By), FVector2D(Bx + Pw + 8 * S, By + Ph + 30 * S));
			const bool bOver = bFree && Box.IsInside(Seen);
			DrawRect(B.pressed ? UiPicked : bOver && B.enabled ? UiOver : UiRow, Bx, By, Pw + 8 * S, Ph + 30 * S);
			if (B.pressed) DrawRect(UiGold, Bx, By + Ph + 28 * S, Pw + 8 * S, 2 * S);
			if (UTexture2D* Shown = Choice(B.picture)) { FCanvasTileItem Tile(FVector2D(Bx + 4 * S, By + 4 * S), Shown->GetResource(), FVector2D(Pw, Ph), FLinearColor(1, 1, 1, B.enabled ? 1 : 0.4f)); Tile.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(Tile); }
			else if (Picture >= 0) Icon(Picture, Bx + 4 * S + (Pw - 64 * S) / 2, By + 16 * S, 64 * S, B.enabled ? 1 : 0.35f);
			FString Name = Label;
			while (Name.Len() > 3 && Wide(Name, 0.85f) > Pw) Name = Name.LeftChop(4) + TEXT("...");
			WriteText(Name, B.enabled ? UiInk : UiDim, Bx + 4 * S + (Pw - Wide(Name, 0.85f)) / 2, By + Ph + 7 * S, Font, 0.85f * S);
			if (*B.badge) if (UTexture2D* Sign = BadgePicture(IconNumber(B.icon), B.badge)) DrawTexture(Sign, Bx + Pw - 30 * S, By + 6 * S, 32 * S, 32 * S, 0, 0, 1, 1, FLinearColor::White, BLEND_Translucent);
			/* What cannot be built yet, or no more, shows its year. The words are in the tip. */
			if (const FString Year = B.enabled ? FString() : YearIn(B.why); !Year.IsEmpty()) { DrawRect(UiBack.CopyWithNewOpacity(0.8f), Bx + 4 * S + (Pw - 60 * S) / 2, By + 38 * S, 60 * S, 26 * S); WriteText(Year, UiGold, Bx + 4 * S + (Pw - Wide(Year)) / 2, By + 42 * S, Font, S); }
			KeyFor(B, Bx + 6 * S, By + 6 * S);
			if (bOver && !Tip.IsEmpty()) TipFor(Tip);
			if (bFree && B.enabled) P.Buttons.Add({Box, ERvAct::Ui, Value});
			Bx += Pw + 14 * S;
			return;
		}
		UTexture2D* const Badged = Picture >= 0 && *B.badge ? BadgePicture(Picture, B.badge) : nullptr;
		if (Picture >= 0 && Label.IsEmpty())
		{
			const float At = Bx;
			IconButton(P, Picture, Tip, Bx, By - 1 * S, S, ERvAct::Ui, Value, B.pressed, B.enabled, 27, Badged);
			KeyFor(B, At + 1 * S, By + 1 * S);
		}
		else
		{
			if (Picture >= 0) { if (Badged) DrawTexture(Badged, Bx, By + 1 * S, 22 * S, 22 * S, 0, 0, 1, 1, FLinearColor(1, 1, 1, B.enabled ? 1 : 0.35f), BLEND_Translucent); else Icon(Picture, Bx, By + 1 * S, 22 * S, B.enabled ? 1 : 0.35f); Bx += 24 * S; }
			Button(P, Label, Bx, By, S, ERvAct::Ui, Value, B.pressed, B.enabled);
			if (FBox2D(FVector2D(From, By), FVector2D(Bx, By + 25 * S)).IsInside(Seen) && !Tip.IsEmpty()) TipFor(Tip);
		}
		Lies(FBox2D(FVector2D(From, By), FVector2D(Bx, By + 25 * S)), rvui::NO_ROW, 0, bInRow ? 0 : B.id, true);
		if (!bFree) P.Buttons.SetNum(Before);
	};
	auto Head = [&](const rvui::Part& Part) {
		if (Part.title.empty() && (Part.kind == rvui::Part::Kind::Buttons || Part.buttons.empty())) return;
		WriteText(Words(Part.title), UiGold, X, Y, Font, 1.05f * S);
		if (Part.kind != rvui::Part::Kind::Buttons && !Part.buttons.empty()) { float Bx = X + Wide(Words(Part.title), 1.05f) + 16 * S; for (const rvui::Button& B : Part.buttons) Press(B, Bx, Y - 4 * S); }
		Y += 26 * S;
	};
	auto Put = [&](const rvui::Cell& C, float Cx, float Cy, float Room, bool bRight, float Size = 1) {
		if (C.share >= 0) DrawRect(UiBar, Cx, Cy + 2 * S, FMath::Clamp(float(C.share), 0.f, 1.f) * (Room - 8 * S), Line - 6 * S);
		float Tx = Cx;
		if (C.colour >= 0) { DrawRect(RvPaintColour(uint8(C.colour + 1)), Tx, Cy + 5 * S, 10 * S, 10 * S); Tx += 14 * S; }
		if (C.face) { DrawFace(*C.face, Tx, Cy, 18 * S); Tx += 23 * S; }
		const int32 Picture = IconNumber(C.icon);
		if (Picture >= 0) { Icon(Picture, Tx, Cy, 20 * S); Tx += 23 * S; }
		FString Text = Said(C.text);
		while (Text.Len() > 3 && Wide(Text, Size) > Room - (Tx - Cx) - 6 * S) Text = Text.LeftChop(4) + TEXT("...");
		const float At = bRight ? Cx + Room - 10 * S - Wide(Text, Size) : Tx;
		WriteText(Text, Colour(C.tone, C.company), At, Cy + 3 * S, Font, Size * S);
		if (!C.tip.empty() && FBox2D(FVector2D(Cx, Cy), FVector2D(Cx + Room, Cy + Line)).IsInside(Seen)) TipFor(Words(C.tip));
	};

	/* The head of the window. */
	{
		float Tx = X;
		if (const int32 Picture = IconNumber(Sheet.icon); Picture >= 0) { Icon(Picture, Tx, Y - 3 * S, 24 * S); Tx += 30 * S; }
		WriteText(Words(Sheet.title), UiGold, Tx, Y, Font, 1.25f * S);
		float A = Left + W - 32 * S;
		const int32 Before = P.Buttons.Num();
		Button(P, TEXT("x"), A, Top + 7 * S, S, ERvAct::Ui, Keep([] { rvui::Act Shut; Shut.close = true; return Shut; }()), false, true);
		if (Sheet.back) { A = Left + W - 96 * S; Button(P, TEXT("Back"), A, Top + 7 * S, S, ERvAct::Ui, Keep(rvui::Go(*Sheet.back), true), false, true); }
		if (!bFree) P.Buttons.SetNum(Before);
		Y += 36 * S;
	}

	for (const rvui::Part& Part : Sheet.parts)
	{
		Head(Part);
		switch (Part.kind)
		{
			case rvui::Part::Kind::Text:
				for (const rvui::Row& R : Part.rows) if (!R.cells.empty())
				{
					const rvui::Cell& C = R.cells[0];
					if (C.picture)
					{
						/* The picture of a page of the story: as wide as the window, but never higher than a part of the screen. */
						if (UTexture2D* Picture = Pane.Ask.window == rvui::Window::Saves ? SavePicture(*P.World, C.key) : StoryPicture(*P.World, uint32(C.key)))
						{
							const float Pw = FMath::Max(1.f, Picture->GetSurfaceWidth()), Ph = FMath::Max(1.f, Picture->GetSurfaceHeight());
							const float Scale = FMath::Min((Right - X) / Pw, 420 * S / Ph);
							DrawTexture(Picture, X + (Right - X - Pw * Scale) / 2, Y, Pw * Scale, Ph * Scale, 0, 0, 1, 1, FLinearColor::White, BLEND_Translucent);
							Y += Ph * Scale + 10 * S;
						}
						continue;
					}
					/* A long text goes on in the next line. */
					const bool bPlain = C.icon[0] == 0 && C.colour < 0 && C.share < 0 && !C.face;
					const TArray<FString> Lines = bPlain ? Wrap(Words(C.text), Right - X, Font, S) : TArray<FString>();
					if (Lines.Num() < 2) { Put(C, X, Y, Right - X, false); Y += 21 * S; continue; }
					for (const FString& Text : Lines) { WriteText(Text, Colour(C.tone, C.company), X, Y + 3 * S, Font, S); Y += 21 * S; }
				}
				break;
			case rvui::Part::Kind::Facts:
			{
				/* A face stands large at the left, with all facts beside it. */
				const rvui::Face* Face = nullptr;
				for (const rvui::Row& R : Part.rows) for (const rvui::Cell& C : R.cells) if (C.face && !Face) Face = &*C.face;
				const float Begin = Y, From = X + (Face ? 118 * S : 0), Names = (Face ? 190 : 250) * S;
				if (Face) DrawFace(*Face, X, Y + 2 * S, 104 * S);
				for (const rvui::Row& R : Part.rows)
				{
					if (R.cells.size() > 0) Put(R.cells[0], From, Y, Names, false);
					if (R.cells.size() > 1)
					{
						if (Face && R.cells[1].face) { rvui::Cell Plain = R.cells[1]; Plain.face.reset(); Put(Plain, From + Names, Y, Right - From - Names, false); }
						else Put(R.cells[1], From + Names, Y, Right - From - Names, false);
						if (bFree && R.cells[1].act) P.Buttons.Add({FBox2D(FVector2D(From + Names, Y), FVector2D(Right, Y + 21 * S)), ERvAct::Ui, Keep(*R.cells[1].act)});
					}
					Y += 21 * S;
				}
				if (Face) Y = FMath::Max(Y, Begin + 138 * S);
				break;
			}
			case rvui::Part::Kind::Buttons:
			{
				float Bx = X;
				bool bTall = false;
				for (const rvui::Button& B : Part.buttons)
				{
					const bool bPicture = B.picture && *B.picture;
					const float Needed = bPicture ? 132 * S : (IconNumber(B.icon) >= 0 ? 30 * S : 0) + (B.text.empty() ? 0 : Wide(Words(B.text)) + 110 * S);
					if (Bx > X && Bx + FMath::Min(Needed, 260 * S) > Right) { Bx = X; Y += (bTall ? 129 : 31) * S; bTall = false; }
					bTall |= bPicture;
					Press(B, Bx, Y);
				}
				Y += (bTall ? 132 : 34) * S;
				break;
			}
			case rvui::Part::Kind::Table:
			{
				/* Each column as wide as its longest text; one of them takes what is left. */
				float Tools = 0;
				for (const rvui::Row& R : Part.rows) Tools = FMath::Max(Tools, R.buttons.size() * 31 * S);
				TArray<float> Widths;
				float Sum = 0;
				int32 Grows = -1;
				for (int32 c = 0; c < int32(Part.columns.size()); c++)
				{
					const rvui::Column& C = Part.columns[c];
					Widths.Add(FMath::Max(Wide(Words(C.widest)), Wide(Words(C.title)) + 14 * S) + 18 * S);
					Sum += Widths.Last();
					if (C.grows && Grows < 0) Grows = c;
				}
				const float Room = Right - X - Tools;
				if (Grows >= 0) Widths[Grows] = FMath::Max(60 * S, Widths[Grows] + Room - Sum);
				else if (Sum > Room) for (float& Each : Widths) Each *= Room / Sum;
				float Cx = X;
				for (int32 c = 0; c < int32(Part.columns.size()); c++)
				{
					const rvui::Column& C = Part.columns[c];
					const FString Title = Said(C.title) + (C.sorted > 0 ? TEXT(" ^") : C.sorted < 0 ? TEXT(" v") : TEXT(""));
					const FBox2D Box(FVector2D(Cx, Y), FVector2D(Cx + Widths[c], Y + Line));
					const bool bOver = bFree && C.act && Box.IsInside(Seen);
					if (bOver) DrawRect(UiOver, Cx, Y, Widths[c] - 2 * S, Line);
					WriteText(Title, C.sorted ? UiGold : UiDim, C.right ? Cx + Widths[c] - 10 * S - Wide(Title) : Cx + 2 * S, Y + 3 * S, Font, S);
					if (bOver && !C.tip.empty()) TipFor(Words(C.tip));
					if (bFree && C.act) P.Buttons.Add({Box, ERvAct::Ui, Keep(*C.act)});
					Cx += Widths[c];
				}
				Y += Line + 2 * S;
				/* As many rows as fit: the library gets that number with the next question. */
				const int32 Fits = FMath::Clamp(FMath::FloorToInt((Floor - Y - 30 * S) / Line), 4, 40);
				if (Fits != Pane.Ask.count) { Pane.Ask.count = Fits; P.SendUi(Index); }
				if (Part.rows.empty()) { WriteText(Words(Part.empty), UiDim, X, Y + 3 * S, Font, S); Y += Line; }
				int32 Shown = 0;
				for (const rvui::Row& R : Part.rows)
				{
					if (Shown++ >= Fits) break;
					const FBox2D Box(FVector2D(X - 4 * S, Y), FVector2D(Right, Y + Line - 1 * S));
					const bool bOver = bFree && Box.IsInside(Seen);
					DrawRect(R.picked ? UiPicked : bOver ? UiOver : Shown % 2 ? UiRow : FLinearColor(0, 0, 0, 0), X - 4 * S, Y, Right - X + 4 * S, Line - 1 * S);
					if (bFree && R.act) P.Buttons.Add({Box, ERvAct::Ui, Keep(*R.act)});
					Lies(Box, R.key, 0);
					Cx = X + R.depth * 16 * S;
					for (int32 c = 0; c < int32(R.cells.size()) && c < Widths.Num(); c++)
					{
						const rvui::Cell& C = R.cells[c];
						const float Room = Widths[c] - (c == 0 ? R.depth * 16 * S : 0);
						Put(C, Cx, Y, Room, Part.columns[c].right || C.measure != rvui::Measure::None);
						if (bFree && C.act) P.Buttons.Add({FBox2D(FVector2D(Cx, Y), FVector2D(Cx + Room, Y + Line - 1 * S)), ERvAct::Ui, Keep(*C.act)});
						Cx += Room;
					}
					float Bx = Right - Tools;
					if (bOver || R.picked) for (const rvui::Button& B : R.buttons) Press(B, Bx, Y - 1 * S, true);
					Y += Line;
				}
				if (Part.total > int32(Part.rows.size()) || Part.from > 0)
				{
					WriteText(FString::Printf(TEXT("%d to %d of %d   (turn the wheel for more)"), Part.from + 1, Part.from + FMath::Min(Fits, int32(Part.rows.size())), Part.total), UiDim, X, Y + 4 * S, Font, 0.9f * S);
					Y += 22 * S;
				}
				Y += 8 * S;
				break;
			}
			case rvui::Part::Kind::Strip:
				for (const rvui::Row& R : Part.rows)
				{
					float Cx = X;
					Lies(FBox2D(FVector2D(X, Y), FVector2D(Right, Y + Line)), R.key, 0);
					for (int32 c = 0; c < int32(R.cells.size()) && Cx < Right - 40 * S; c++)
					{
						const rvui::Cell& C = R.cells[c];
						if (C.gap)
						{
							/* Wider while something is dragged, so that the mouse finds it. */
							const float Gap = (P.Dragging() ? 16 : 5) * S;
							Lies(FBox2D(FVector2D(Cx, Y), FVector2D(Cx + Gap, Y + Line)), R.key, C.key);
							Cx += Gap;
							continue;
						}
						const float Room = c == 0 ? 150 * S : FMath::Max(34 * S, Wide(Words(C.text)) + (IconNumber(C.icon) >= 0 ? 34 : 14) * S);
						if (c > 0) DrawRect(C.picked ? UiPicked : UiRow, Cx, Y, Room - 3 * S, Line - 2 * S);
						Put(C, Cx + 2 * S, Y, Room, false, c == 0 ? 1 : 0.9f);
						if (bFree && C.act) P.Buttons.Add({FBox2D(FVector2D(Cx, Y), FVector2D(Cx + Room - 3 * S, Y + Line - 2 * S)), ERvAct::Ui, Keep(*C.act)});
						if (C.key) Lies(FBox2D(FVector2D(Cx, Y), FVector2D(Cx + Room, Y + Line)), R.key, C.key);
						Cx += Room;
					}
					Y += Line + 2 * S;
				}
				Y += 6 * S;
				break;
			case rvui::Part::Kind::Graph:
			{
				/* Lines or bars between the lowest and the highest value. */
				const float Gh = 150 * S, Gw = Right - X - 150 * S;
				double Low = 0, Top2 = 1;
				for (const rvui::Line& L : Part.lines) for (const double V : L.values) if (V == V) { Low = FMath::Min(Low, V); Top2 = FMath::Max(Top2, V); }
				DrawRect(UiRow, X, Y, Gw, Gh);
				int32 Number = 0;
				for (const rvui::Line& L : Part.lines)
				{
					const FLinearColor Is = L.company ? RvPaintColour(L.company) : Colour(L.tone, 0);
					const int32 N = int32(L.values.size());
					for (int32 i = 0; i < N; i++)
					{
						if (L.values[i] != L.values[i]) continue;
						const float Px = X + Gw * (i + 0.5f) / FMath::Max(N, 1), Py = Y + Gh - Gh * float((L.values[i] - Low) / (Top2 - Low));
						if (Part.bars) DrawRect(Is, Px - 3 * S, Py, 6 * S, Y + Gh - Py);
						else if (i > 0 && L.values[i - 1] == L.values[i - 1]) Canvas->K2_DrawLine(FVector2D(X + Gw * (i - 0.5f) / N, Y + Gh - Gh * float((L.values[i - 1] - Low) / (Top2 - Low))), FVector2D(Px, Py), 2 * S, Is);
					}
					DrawRect(Is, X + Gw + 12 * S, Y + (4 + Number * 20) * S, 10 * S, 10 * S);
					WriteText(Words(L.name), UiInk, X + Gw + 28 * S, Y + Number * 20 * S, Font, 0.9f * S);
					Number++;
				}
				Y += Gh + 10 * S;
				break;
			}
			case rvui::Part::Kind::View:
			{
				/* The land through a camera of its own. */
				const float Vh = (Right - X) * 9 / 16;
				const FBox2D Box(FVector2D(X, Y), FVector2D(Right, Y + Vh));
				bool bHides = Y + 40 * S > Canvas->ClipY || Right < 0 || X > Canvas->ClipX;
				for (int32 i = Index + 1; i < P.Panes.Num(); i++) bHides |= P.Panes[i].Box.bIsValid && P.Panes[i].Box.IsInside(Box.Min + FVector2D(1, 1)) && P.Panes[i].Box.IsInside(Box.Max - FVector2D(1, 1));
				DrawView(P, Slot, Part, Box, bHides);
				Y += Vh + 10 * S;
				break;
			}
			default: break;
		}
	}
	High = FMath::Clamp(Y - Top + 6 * S, 120 * S, Floor - Top + 40 * S);

	/* The small window that asks for something before a button can do its work. */
	if (!P.bUiAsked || P.UiAskedSlot != Slot || P.OnMap()) return true;
	const rvui::Input& In = P.UiAsked.input;
	const int32 Count = int32(In.options.size()), Columns = In.need == rvui::Need::Pick ? FMath::Max(1, (Count + 13) / 14) : 1, PerColumn = (Count + Columns - 1) / Columns;
	const float Aw = (In.need == rvui::Need::Pick ? 30 + Columns * 210 : 420) * S, Ah = (In.need == rvui::Need::Pick ? 86 + PerColumn * 28 : 124) * S;
	const float Ax = Left + (W - Aw) / 2, Ay = Top + 90 * S;
	if (Ay + Ah + 10 * S > Top + High) DrawRect(UiBack, Left, Top + High, W, Ay + Ah + 10 * S - Top - High); // A short window grows under the question.
	DrawRect(UiShade, Left, Top, W, High);
	DrawRect(UiBack.CopyWithNewOpacity(0.97f), Ax, Ay, Aw, Ah);
	DrawRect(UiGold, Ax, Ay, Aw, 2 * S);
	const FString Question = In.question.empty() ? Words(P.UiAsked.tip) : Words(In.question);
	WriteText(Question, UiGold, Ax + 14 * S, Ay + 12 * S, Font, 1.05f * S);
	float Bx = Ax + 14 * S;
	const float By = Ay + Ah - 36 * S;
	switch (In.need)
	{
		case rvui::Need::Pick:
			for (int32 i = 0; i < Count; i++)
			{
				const rvui::Option& O = In.options[i];
				float Ox = Ax + (14 + (i / PerColumn) * 210) * S;
				const float Oy = Ay + (42 + (i % PerColumn) * 28) * S;
				if (O.colour >= 0) { DrawRect(RvPaintColour(uint8(O.colour + 1)), Ox, Oy + 6 * S, 12 * S, 12 * S); Ox += 16 * S; }
				if (const int32 Picture = IconNumber(O.icon); Picture >= 0) { Icon(Picture, Ox, Oy + 1 * S, 22 * S, O.enabled ? 1 : 0.35f); Ox += 25 * S; }
				const float From = Ox;
				Button(P, O.text.empty() ? FString::Printf(TEXT("%lld"), (long long)O.value) : Words(O.text), Ox, Oy, S, ERvAct::UiGive, i, O.now, O.enabled);
				if (!O.enabled && !O.why.empty() && FBox2D(FVector2D(From, Oy), FVector2D(Ox, Oy + 25 * S)).IsInside(Seen)) TipFor(Words(O.why));
			}
			Button(P, TEXT("Cancel"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		case rvui::Need::Text:
			DrawRect(UiRow, Ax + 14 * S, Ay + 44 * S, Aw - 28 * S, 28 * S);
			WriteText(RvAsIs(P.UiTyped + (FMath::Fmod(FPlatformTime::Seconds(), 1.0) < 0.5 ? TEXT("|") : TEXT(" "))), UiInk, Ax + 22 * S, Ay + 49 * S, Font, S);
			Button(P, TEXT("Ready (Enter)"), Bx, By, S, ERvAct::UiGive, -2, false, true);
			Button(P, TEXT("Cancel (Esc)"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		case rvui::Need::Number:
		{
			float Nx = Ax + 14 * S;
			Button(P, TEXT("-"), Nx, Ay + 46 * S, S, ERvAct::UiGive, -3, false, P.UiNumber > In.least);
			const FString Shown = Words(rvui::TextOf(In, P.UiNumber));
			WriteText(Shown, UiInk, Nx + 6 * S, Ay + 50 * S, Font, 1.1f * S);
			Nx += Wide(Shown, 1.1f) + 20 * S;
			Button(P, TEXT("+"), Nx, Ay + 46 * S, S, ERvAct::UiGive, -4, false, P.UiNumber < In.most);
			Button(P, TEXT("Ready"), Bx, By, S, ERvAct::UiGive, -2, false, true);
			Button(P, TEXT("Cancel"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		}
		case rvui::Need::Key:
			WriteText(TEXT("Press the key, alone or with Ctrl, Shift or Alt"), UiDim, Ax + 14 * S, Ay + 46 * S, Font, S);
			Button(P, TEXT("Cancel (Esc)"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		case rvui::Need::Sure:
			Button(P, TEXT("Yes"), Bx, By, S, ERvAct::UiGive, -2, false, true);
			Button(P, TEXT("No"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
		default:
			WriteText(TEXT("Clicking on the map for this comes in a later version."), UiDim, Ax + 14 * S, Ay + 46 * S, Font, S);
			Button(P, TEXT("Cancel"), Bx, By, S, ERvAct::UiGive, -1, false, true);
			break;
	}
	return true;
}
